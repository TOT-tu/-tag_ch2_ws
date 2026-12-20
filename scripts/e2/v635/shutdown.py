"""Only the observed SLAM invalid-context shutdown signature is eligible."""
import re
from decimal import Decimal


def audit(log, bridge_exit, trace, end, sent):
    deaths = [i for i,line in enumerate(log) if 'process has died' in line]
    if not deaths:
        return 'PASS'
    if len(deaths)!=1 or any(x.get('action')=='SIGKILL' for x in trace):
        raise ValueError('multiple deaths or forced cleanup')
    death, = deaths
    match = re.search(r"\[(async_slam_toolbox_node-\d+)\]: process has died \[pid (\d+), exit code -6, cmd '/[^ ]*/slam_toolbox/async_slam_toolbox_node ",log[death])
    if not match:
        raise ValueError('unapproved death')
    node,pid = match.groups()
    if not any(m['pid']==int(pid) and m['state']!='Z' for m in end['members']):
        raise ValueError('SLAM absent before group shutdown')
    start, = [i for i,l in enumerate(log) if f'[{node}]: process started with pid [{pid}]' in l]
    signal, = [i for i,l in enumerate(log) if l.startswith(f'[{node}]') and 'signal_handler(SIGINT/SIGTERM)' in l]
    abort, = [i for i,l in enumerate(log) if 'terminate called' in l]
    if not (start < bridge_exit < signal < abort < death
            and log[abort].startswith(f'[{node}]') and 'std::runtime_error' in log[abort]
            and log[abort+1].startswith(f'[{node}]')
            and log[abort+1].endswith("context cannot be slept with because it's invalid")):
        raise ValueError('shutdown signature/order')
    stamp = re.search(r'\[(\d+\.\d+)\]',log[signal])
    if not stamp or Decimal(stamp[1])*10**9 <= sent:
        raise ValueError('signal timestamp')
    for idx,line in enumerate(log[:death]):
        # Some image transports log a final publish after their own signal.
        image = re.fullmatch(r'\[(image_bridge-\d+)\] \[FATAL\] \[(\d+\.\d+)\] \[ros_gz_image\]: Call to publish\(\) on an invalid image_transport::Publisher',line)
        if image:
            tag,when=image.groups()
            pid_image,=[l.split('pid [')[1].split(']')[0] for l in log[:bridge_exit]
                        if f'[{tag}]: process started with pid [' in l]
            stop,=[l for l in log[bridge_exit:idx] if l.startswith(f'[{tag}]') and 'signal_handler(SIGINT/SIGTERM)' in l]
            stamp_image=re.search(r'\[(\d+\.\d+)\]',stop)
            if (stamp_image and Decimal(when)>=Decimal(stamp_image[1])>Decimal(sent)/10**9
                    and any(f'[{tag}]: process has finished cleanly [pid {pid_image}]' in l for l in log[idx+1:])):
                print('WARN_IMAGE_AFTER_SIGNAL',tag,when,file=__import__('sys').stderr)
                continue
        # Recovered candidate and preemption diagnostics require separate UUID and Oracle checks.
        known = (('[planner_server-' in line and 'Failed to create a plan from potential when a legal potential was found.' in line)
                 or ('[bt_navigator-' in line and line.endswith('Failed to get result for follow_path in node halt!')))
        if ('[ERROR]' in line and not known) or '[FATAL]' in line or 'Traceback' in line:
            raise ValueError('runtime fault')
    return 'WARN_SLAM_SHUTDOWN_RAW_FAIL_MINUS6'
